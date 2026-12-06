export type Role = 'ADMIN' | 'ORGANIZER' | 'ATTENDEE' | 'STAFF';

export type EventStatus = 'DRAFT' | 'PUBLISHED' | 'ONGOING' | 'COMPLETED' | 'CANCELLED';

export interface User {
  id: number;
  name: string;
  email: string;
  role: Role;
  organization?: string;
  bio?: string;
  phone?: string;
  isActive?: boolean;
  createdAt?: string;
  registrationCount?: number;
}

export interface TicketTier {
  id: number;
  name: string;
  description: string;
  price: number;
  quantityTotal: number;
  quantitySold: number;
  available: number;
}

export interface EventItem {
  id: number;
  title: string;
  slug: string;
  description: string;
  category: string;
  status: EventStatus;
  organizerId: number;
  organizerName: string;
  venueId: number;
  venueName: string;
  venueLocation: string;
  venueAddress?: string;
  venueCapacity: number;
  speakerName: string;
  resources: string[];
  startTime: string;
  endTime: string;
  maxCapacity: number;
  imageUrl: string;
  isFeatured: boolean;
  createdAt: string;
  totalSold: number;
  spotsRemaining: number;
  minPrice?: number;
  waitlistCount: number;
  tiers: TicketTier[];
  myRegistration?: { id: number; qrCode: string; status: string };
  myWaitlist?: { id: number; position: number };
}

export interface Venue {
  id: number;
  name: string;
  location: string;
  address: string;
  capacity: number;
  amenities: string[];
  hourlyRate: number;
  description: string;
  imageUrl: string;
  isActive: boolean;
  eventCount: number;
}

export interface Registration {
  id: number;
  eventId: number;
  eventTitle: string;
  eventCategory: string;
  eventStatus: EventStatus;
  startTime: string;
  endTime: string;
  imageUrl: string;
  venueName: string;
  venueLocation: string;
  tierName: string;
  status: 'CONFIRMED' | 'CANCELLED';
  unitPrice: number;
  discountAmount: number;
  totalPaid: number;
  qrCode: string;
  registeredAt: string;
  cancelledAt?: string;
  checkedIn: boolean;
  checkedInAt?: string;
  checkinMethod?: string;
}

export interface WaitlistEntry {
  id: number;
  eventId: number;
  eventTitle: string;
  startTime: string;
  venueName: string;
  tierName: string;
  position: number;
  status: 'WAITING' | 'PROMOTED' | 'CANCELLED';
  createdAt: string;
}

export interface NotificationItem {
  id: number;
  title: string;
  message: string;
  type: 'INFO' | 'SUCCESS' | 'WARNING' | 'PROMOTION';
  isRead: boolean;
  link: string;
  createdAt: string;
}

export interface AuditLog {
  id: number;
  userId: number | null;
  userEmail: string;
  action: string;
  entityType: string;
  entityId: number;
  details: Record<string, unknown>;
  ipAddress: string;
  createdAt: string;
}

export interface AnalyticsData {
  summary: {
    totalEvents: number;
    publishedEvents: number;
    ongoingEvents: number;
    completedEvents: number;
    totalRegistrations: number;
    totalCheckins: number;
    checkinRate: number;
    totalRevenue: number;
    totalWaitlist: number;
  };
  byCategory: { category: string; registrations: number; revenue: number }[];
  topEvents: {
    id: number;
    title: string;
    category: string;
    status: EventStatus;
    maxCapacity: number;
    registrations: number;
    revenue: number;
    checkins: number;
  }[];
  regTimeline: { date: string; count: number; revenue: number }[];
  venueStats: { id: number; name: string; capacity: number; eventCount: number }[];
}

export interface RecommendationItem {
  id: number;
  title: string;
  description: string;
  category: string;
  status: EventStatus;
  startTime: string;
  endTime: string;
  maxCapacity: number;
  imageUrl: string;
  venueName: string;
  venueLocation: string;
  totalSold: number;
  spotsRemaining: number;
  minPrice: number;
  reason: string;
  matchScore: number;
}
